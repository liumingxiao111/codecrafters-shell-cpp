#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <unistd.h>
#include <sys/wait.h>

std::vector<std::string> tokenize(const std::string& str, const char& delimiters) {
	auto tmp = str;
	tmp.push_back(delimiters);
	std::vector<std::string> tokens;
	size_t start = 0, len = tmp.size();

	bool Single_Quotes = false;
	bool Delimiters = true;

	for (int i = 0; i < len; i++){
		if(tmp[i]=='\''){
			if(Single_Quotes){
				Single_Quotes = false;
				if(i != start){
					if(Delimiters){
						tokens.push_back(tmp.substr(start, i - start));
					}
					else{
						tokens.back()+=tmp.substr(start, i - start);
					}
					Delimiters=false;
				}
				start = i + 1;
			}
			else{
				if(Delimiters){
					tokens.push_back(tmp.substr(start, i - start));
				}
				else{
					tokens.back()+=tmp.substr(start, i - start);
				}
				Delimiters = false;
				Single_Quotes = true;
				start = i + 1;
			}
			continue;
		}
		if(!Single_Quotes){
			if (tmp[i] == delimiters){
				if(i != start){
					if(Delimiters){
						tokens.push_back(tmp.substr(start, i - start));
					}
					else{
						tokens.back()+=tmp.substr(start, i - start);
					}
				}
				start = i + 1;
				Delimiters = true;
			}
		}
	}
	// std::cout<<tokens.size()<<std::endl;
	// for (int i = 0; i < tokens.size(); i++) {
	// 	std::cout << tokens[i] << 3;
	// }
	return tokens;
}

int main() {
	// Flush after every std::cout / std:cerr
	std::cout << std::unitbuf;
	std::cerr << std::unitbuf;

	std::string input;

	while (1) {
		std::cout << "$ ";
		std::getline(std::cin, input);

		auto res = tokenize(input, ' ');

		if (res[0] == "echo") {
			for (int i = 1; i < res.size(); i++) {
				std::cout << res[i] << ((i == res.size() - 1) ? '\n' : ' ');
			}
		}
		else if (res[0] == "exit") {
			break;
		}
		else if (res[0] == "pwd") {
			std::filesystem::path currentDir = std::filesystem::current_path();
			std::cout << currentDir.string() << std::endl;
		}
		else if (res[0] == "cd") {
			if(res[1] == "~") {
				const char* path = std::getenv("HOME");
				std::filesystem::current_path(path);
			}
			else if (std::filesystem::exists(res[1])) {
				std::filesystem::current_path(res[1]);
			}
			else {
				std::cout<<"cd: "<<res[1]<<": No such file or directory"<<std::endl;
			}
		}
		else if (res[0] == "type") {
			if (res[1] == "echo" || res[1] == "cd" || res[1] == "exit" || res[1] == "type" || res[1] == "pwd") {
				std::cout << res[1] << " is a shell builtin" << std::endl;
			}
			else {
				const char* path = std::getenv("PATH");
				auto paths = tokenize(path, ':');
				bool is_find = false;

				for (const auto& p : paths) {
					std::filesystem::path full = std::filesystem::path(p) / res[1];

					if (access(full.c_str(), X_OK) == 0) {
						is_find = true;
						std::cout << res[1] << " is " << full.string() << std::endl;
						break;
					}
				}
				if (!is_find) {
					std::cout << res[1] << ": not found" << std::endl;
				}
			}
		}
		else {

			const char* path = std::getenv("PATH");
			auto paths = tokenize(path, ':');
			bool is_find = false;

			for (const auto& p : paths) {
				std::filesystem::path full = std::filesystem::path(p) / res[0];
				if (access(full.c_str(), X_OK) == 0) {
					is_find = true;

					pid_t pid = fork();
    				if (pid == 0) {
    				    std::vector<char*> cargs;
						
						for (int i = 0; i < res.size(); i++) {
							cargs.push_back((char*)res[i].c_str());
						}
    				    
						cargs.push_back(nullptr);
    				    execv(full.c_str(), cargs.data());

    				} 
					else {
						int status;
    				    waitpid(pid, &status, 0);    
					} 

					break;
				}
			}

			if(!is_find){
				for (int i = 0; i < res.size(); i++) {
					std::cout << res[i] << ((i == res.size() - 1) ? '\0' : ' ');
				}
				std::cout << ": command not found" << std::endl;
			}
		}
	}

	return 0;
}
